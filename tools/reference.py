#!/usr/bin/env python3
"""Index a local reference folder and make silent contact sheets or frame sequences."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

VIDEO = {'.mp4', '.mov', '.mkv', '.webm', '.m4v', '.avi'}
ROOT = Path(__file__).resolve().parents[1] / 'Local'
CACHE_FORMAT = 1


def seconds(value):
    result = 0.0
    for part in value.split(':'):
        result = result * 60 + float(part)
    if not 0 <= result < 1e8:
        raise argparse.ArgumentTypeError('Invalid time')
    return result


def stamp(path):
    info = path.stat()
    return [info.st_size, info.st_mtime_ns]


def save(path, data):
    tmp = path.with_suffix('.tmp')
    tmp.write_text(json.dumps(data, ensure_ascii=False, indent=2)+'\n', encoding='utf8')
    tmp.replace(path)


def render(path, folder, start, duration, every, frames):
    name = 'frame' if frames else 'sheet'
    csv_path = folder/'times.csv'
    if (folder/'done.json').is_file() and csv_path.is_file():
        count = json.loads((folder/'done.json').read_text())['files']
        if len(list(folder.glob(name+'-*.jpg'))) == count:
            return False
    if not shutil.which('ffmpeg'):
        raise RuntimeError('Для видео нужен FFmpeg. Установите его командой brew install ffmpeg.')
    folder.mkdir(parents=True, exist_ok=True)
    filters = []
    if duration:
        filters.append(f'trim=duration={duration}')
    if not frames:
        filters += [f"select='isnan(prev_selected_t)+gte(t-prev_selected_t,{every})'",
                    'scale=320:180:force_original_aspect_ratio=decrease',
                    'pad=320:180:(ow-iw)/2:(oh-ih)/2']
    filters.append('showinfo')
    if not frames:
        filters.append('tile=4x4:padding=2:margin=2')
    with tempfile.TemporaryDirectory(dir=folder) as scratch:
        out = Path(scratch)
        cmd = ['ffmpeg','-nostdin','-hide_banner','-nostats','-ss',str(start),
               '-protocol_whitelist','file','-i',str(path),'-map','0:v:0','-an','-sn','-dn',
               '-vf',','.join(filters),'-fps_mode','passthrough','-q:v','3',
               str(out/(name+'-%07d.jpg'))]
        with (out/'times.csv').open('w', newline='') as table, subprocess.Popen(
                cmd,stderr=subprocess.PIPE,text=True,errors='replace') as process:
            writer = csv.writer(table)
            writer.writerow(['seconds','jpeg','cell_1_to_16'])
            n = 0
            errors = []
            for line in process.stderr:
                if 'showinfo' not in line:
                    errors = (errors+[line.strip()])[-6:]
                    continue
                match = re.search(r'\bpts_time:\s*([-+.eE0-9]+)',line)
                if match:
                    file_no = n+1 if frames else n//16+1
                    writer.writerow([f'{start+float(match[1]):.6f}', f'{name}-{file_no:07d}.jpg',
                                     '' if frames else 1+n%16])
                    n += 1
            if process.wait() or not n:
                raise RuntimeError('Нет кадров. Проверьте файл и интервал. '+' '.join(errors))
        count = n if frames else (n+15)//16
        if len(list(out.glob('*.jpg'))) != count:
            raise RuntimeError('Не совпало число изображений и меток времени')
        for item in out.iterdir():
            item.replace(folder/item.name)
        save(folder/'done.json',{'frames':n, 'files':count})
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,default=ROOT,help='Folder containing Inbox/')
    parser.add_argument('--video',help='Name relative to Inbox, including extension')
    parser.add_argument('--every',type=seconds,default=5,help='Seconds between thumbnails')
    parser.add_argument('--start',type=seconds,default=0,help='Seconds or HH:MM:SS.s')
    parser.add_argument('--duration',type=seconds,help='Seconds to decode')
    parser.add_argument('--frames',action='store_true',help='All frames at native resolution')
    parser.add_argument('--index-only',action='store_true')
    args = parser.parse_args()
    if not args.every or args.duration == 0 or (args.frames and not args.video):
        parser.error('Use positive intervals. --frames requires --video.')
    root = args.root.resolve()
    inbox = root/'Inbox'
    inbox.mkdir(exist_ok=True,parents=True)
    index = root/'Index.json'
    prior = json.loads(index.read_text(encoding='utf8')) if index.exists() else {}
    items = {}
    for path in sorted(inbox.rglob('*')):
        rel = path.relative_to(inbox)
        if path.is_symlink() or any(s.startswith('.') for s in rel.parts) or not path.is_file():
            continue
        key = rel.as_posix()
        meta = stamp(path)
        items[key] = prior.get(key,{}) if prior.get(key,{}).get('stamp') == meta else {'stamp':meta}
    if args.video and (args.video not in items or Path(args.video).suffix.lower() not in VIDEO):
        parser.error('Видео не найдено в Inbox')
    changed = [k for k,v in items.items() if prior.get(k)!=v]
    removed = sorted(prior.keys()-items.keys())
    if changed or removed or not index.exists():
        save(root/'Changes.json',{'new_or_updated':changed, 'removed':removed})
        save(index, items)
    print(f'Файлов {len(items)}, новых или изменённых {len(changed)}, удалённых {len(removed)}.')
    if args.index_only:
        return
    for key, entry in items.items():
        if Path(key).suffix.lower() not in VIDEO or (args.video and key!=args.video):
            continue
        signature = [CACHE_FORMAT,key,entry['stamp'],args.start,args.duration,
                     'frames' if args.frames else args.every]
        token = hashlib.sha256(json.dumps(signature).encode()).hexdigest()[:20]
        folder = root/'Cache'/token
        if render(inbox/key,folder,args.start,args.duration,args.every,args.frames):
            print('Готово',key,folder)
        else:
            print('Уже обработано',key,folder)
        entry.setdefault('views',{})[token] = {'start':args.start,'duration':args.duration,
            'every':None if args.frames else args.every,'timeline':f'Cache/{token}/times.csv'}
        save(index,items)


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError,OSError) as error:
        sys.exit(str(error))
