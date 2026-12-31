import hashlib
import json
import os
import re
import sys

root = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'apps')
COLORS = ('white', 'green', 'blue', 'red', 'amber')
KINDS = ('tools', 'money', 'fitness', 'games', 'travel', 'radio', 'other')
OLD_MOST = 8000
MOST = 32000


def read(path):
    with open(path, 'rb') as f:
        data = f.read(65537)
    app = os.path.basename(path)[:-4]
    if not re.fullmatch(r'[a-z0-9]{1,16}', app):
        raise ValueError('the file name may use only a-z and 0-9, up to 16')
    if len(data) > 65536:
        raise ValueError('it is over 64 KB')
    if b'\r' in data:
        raise ValueError('use plain line endings (LF), not Windows ones')
    try:
        text = data.decode('ascii')
    except UnicodeDecodeError:
        raise ValueError('use only plain English letters and signs (ASCII)')
    head = {}
    for line in text[:600].split('\n'):
        m = re.fullmatch(r'-- (\w+): (.*\S)', line)
        if not m:
            break
        head[m[1]] = m[2]
    for k in ('name', 'about', 'version', 'api', 'color', 'kind', 'author'):
        if k not in head:
            raise ValueError(f'the header has no "-- {k}:" line')
    if len(head['name']) > 14 or len(head['about']) > 64 or '|' in head['name'] + head['about'] or not (head['name'] + head['about']).isprintable():
        raise ValueError('name has up to 14 characters, about up to 64, and neither has a |')
    if not re.fullmatch(r'[1-9]\d{0,5}', head['version']) or head['api'] != '1':
        raise ValueError('version is a whole number from 1, api is 1')
    if head['color'] not in COLORS:
        raise ValueError('color is one of: ' + ', '.join(COLORS))
    if head['kind'] not in KINDS:
        raise ValueError('kind is one of: ' + ', '.join(KINDS))
    if not re.fullmatch(r'[A-Za-z0-9](?:-?[A-Za-z0-9]){0,38}', head['author']):
        raise ValueError('author is your GitHub user name')
    return {'id': app, 'name': head['name'], 'about': head['about'], 'version': int(head['version']), 'api': 1, 'color': head['color'],
            'kind': head['kind'], 'author': head['author'], 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()}


def everything():
    out = []
    for name in os.listdir(root):
        if name.endswith('.lua'):
            try:
                out.append(read(os.path.join(root, name)))
            except ValueError as e:
                raise SystemExit(f'{name}: {e}')
    return sorted(out, key=lambda a: (a['name'].upper(), a['id']))


def files():
    apps = everything()
    old = new = ''
    for a in apps:
        start = f"{a['id']} {a['version']} {a['api']} {a['size']} {a['sha256']} {a['color']}"
        text = f"{a['name']}|{a['about']}".upper()
        line = f'{start} {text}\n'
        if len(old) + len(line) <= OLD_MOST:
            old += line
        new += f"{start} {a['kind'].upper()} {text}|{a['author'].upper()}\n"
    if len(new) > MOST or len(apps) > 120:
        raise SystemExit('too many apps for the watch: raise ITEMS_MAX and INDEX_MOST first')
    return {'index.txt': old, 'list.txt': new, 'catalog.json': json.dumps(apps, indent=1) + '\n'}


def stale():
    bad = []
    for name, text in files().items():
        path = os.path.join(root, name)
        if not os.path.exists(path) or open(path, newline='').read() != text:
            bad.append(name)
    return bad


if __name__ == '__main__':
    if '--check' in sys.argv:
        bad = stale()
        sys.exit(f"apps/{bad[0]} is out of date: run tools/apps.py" if bad else 0)
    for name, text in files().items():
        with open(os.path.join(root, name), 'w', newline='\n') as f:
            f.write(text)
    print(files()['list.txt'], end='')
