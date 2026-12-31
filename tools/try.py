import argparse
import concurrent.futures
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import zlib

import apps

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = os.path.join(root, 'src')
FLAGS = ['-DLUA_32BITS=1', '-DLUAI_MAXCCALLS=60', '-Icomponents/face', '-Icomponents/run', '-Icomponents/lua']
W, H = 410, 502


def compiler(*args):
    subprocess.run([sys.executable, '-m', 'ziglang', 'cc', '-O1', '-w', *FLAGS, *args], cwd=src, check=True)


def tester(out):
    os.makedirs(out, exist_ok=True)
    code = [f'components/lua/{os.path.basename(f)}' for f in glob.glob(src + '/components/lua/*.c')]
    code += ['components/face/gfx.c', 'components/face/ui.c', 'components/run/run.c', 'host/apps.c']
    objects = [os.path.join(out, os.path.basename(f)[:-2] + '.o') for f in code]
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        list(pool.map(lambda p: compiler('-c', p[0], '-o', p[1]), zip(code, objects)))
    exe = os.path.join(out, 'apps.exe')
    compiler(*objects, '-lm', '-o', exe)
    return exe


def picture(raw):
    data = struct.unpack(f'<{W * H}H', open(raw, 'rb').read(W * H * 2))
    rows = []
    for y in range(H):
        t = min(max(0, 84 - y, y - H + 85), 84)
        k = int(84 - (84 * 84 - t * t) ** .5) if t else 0
        row = bytearray(W * 4 + 1)
        for x in range(k, W - k):
            v = data[y * W + x]
            row[1 + 4 * x:5 + 4 * x] = bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31, 255))
        rows.append(bytes(row))

    def part(name, body):
        return struct.pack('>I', len(body)) + name + body + struct.pack('>I', zlib.crc32(name + body))
    return b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 6, 0, 0, 0)) + part(b'IDAT', zlib.compress(b''.join(rows), 9)) + part(b'IEND', b'')


def play(exe, files, out):
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    files = [os.path.abspath(f).replace('\\', '/') for f in files]
    done = subprocess.run([exe, out, *files], cwd=src, capture_output=True, timeout=480)
    return done.returncode, done.stdout.decode('ascii', 'replace').splitlines()


def rules(path, user):
    a = apps.read(path)
    old = os.path.join(apps.root, a['id'] + '.lua')
    others = [b for b in apps.everything() if b['id'] != a['id']]
    screens = re.findall(r'\{"([^"]+)",S_\w+,C_', open(src + '/components/face/ui.c').read())
    if a['name'].upper() in [b['name'].upper() for b in others] + screens:
        raise ValueError('another app already has this name')
    if user and a['author'].lower() != user.lower():
        raise ValueError(f'author has to be the person who sends it in: {user}')
    if user and os.path.exists(old):
        b = apps.read(old)
        if b['author'].lower() != user.lower():
            raise ValueError(f"this app belongs to {b['author']}. Pick another file name")
        if a['version'] <= b['version']:
            raise ValueError(f"raise its version above {b['version']}")
    return a


def main():
    p = argparse.ArgumentParser(description='Tests one app the way the store does.')
    p.add_argument('app')
    p.add_argument('--user', help='GitHub name of the sender')
    p.add_argument('--out', default=os.path.join(root, 'build-try'))
    o = p.parse_args()
    out = os.path.abspath(o.out)
    try:
        a = rules(o.app, o.user)
    except ValueError as e:
        sys.exit(f'{os.path.basename(o.app)}: {e}')
    raw = os.path.join(out, 'raw')
    try:
        code, lines = play(tester(os.path.join(out, 'obj')), [o.app], raw)
    except subprocess.TimeoutExpired:
        sys.exit(f"{a['id']}: too slow. It did not finish 500 taps in 8 minutes")
    for line in lines:
        print(line)
    for f in glob.glob(raw + '/*.raw'):
        name = re.sub(r'^\w+?0', a['id'], os.path.basename(f)[:-4])
        with open(os.path.join(out, name + '.png'), 'wb') as g:
            g.write(picture(f))
    print('PASSED' if not code else 'NOT PASSED: fix the lines above', '- pictures are in', o.out)
    sys.exit(code)


if __name__ == '__main__':
    main()
