import glob
import json
import os
import re
import shutil
import sys

import apps
import importlib

check = importlib.import_module('try')


def letters():
    code = open(check.src + '/components/face/gfx.c').read()
    table = code[code.index('static const char *GL('):code.index('static float gw(')]
    out = {}
    for m in re.finditer(r"((?:case '[A-Z0-9.,:!?/%+&()\-]':)+)return\"([^\"]+)\"", table):
        for c in re.findall(r"case '(.)'", m[1]):
            out[c] = m[2]
    return out


def main(out):
    out = os.path.abspath(out)
    work = os.path.join(check.root, 'build-try')
    shutil.rmtree(out, ignore_errors=True)
    shutil.copytree(os.path.join(check.root, 'site'), out)
    os.makedirs(os.path.join(out, 'pics'))
    listed = apps.everything()
    files = [os.path.join(apps.root, a['id'] + '.lua') for a in listed]
    raw = os.path.join(work, 'raw')
    code, lines = check.play(check.tester(os.path.join(work, 'obj')), files, raw)
    if code:
        print('\n'.join(lines))
        sys.exit('an app failed its test')
    for i, a in enumerate(listed):
        shots = glob.glob(f'{raw}/play{i + 2}.raw') or [f'{raw}/app{i}.raw']
        with open(f"{out}/pics/{a['id']}.png", 'wb') as f:
            f.write(check.picture(shots[0]))
    with open(out + '/data.js', 'w', newline='\n') as f:
        f.write(f'const APPS = {json.dumps(listed)};\nconst LETTERS = {json.dumps(letters())};\n')
    print(len(listed), 'apps in', out)


if __name__ == '__main__':
    main(sys.argv[1])
