import hashlib
import os
import re
import sys

root = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'apps')
COLORS = ('white', 'green', 'blue', 'red', 'amber')


def index():
    lines = []
    for name in sorted(os.listdir(root)):
        if not name.endswith('.lua'):
            continue
        app = name[:-4]
        with open(os.path.join(root, name), 'rb') as f:
            data = f.read()
        head = dict(re.findall(r'^-- (\w+): (.+)$', data[:600].decode('ascii'), re.M))
        ok = re.fullmatch(r'[a-z0-9]{1,16}', app) and len(head['name']) <= 14 and len(head['about']) <= 64 and '|' not in head['name']
        if not ok or head['color'] not in COLORS or len(data) > 65536 or b'\r' in data:
            raise SystemExit(f'{name}: check its header, size and line endings')
        text = f"{head['name']}|{head['about']}".upper()
        lines.append(f"{app} {int(head['version'])} {int(head['api'])} {len(data)} {hashlib.sha256(data).hexdigest()} {head['color']} {text}\n")
    return ''.join(lines)


if __name__ == '__main__':
    path = os.path.join(root, 'index.txt')
    if '--check' in sys.argv:
        with open(path, newline='') as f:
            sys.exit(0 if f.read() == index() else 'apps/index.txt is out of date: run tools/apps.py')
    with open(path, 'w', newline='\n') as f:
        f.write(index())
    print(index(), end='')
