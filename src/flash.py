import argparse
import os
import struct
import subprocess
import sys
import tempfile

ap = argparse.ArgumentParser(description='Writes a build to the Ommatidion slot in use. Nothing else on the watch is touched.')
ap.add_argument('port')
ap.add_argument('--image', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'watch_os.bin'))
a = ap.parse_args()


def tool(*args):
    r = subprocess.run([sys.executable, '-m', 'esptool', '--chip', 'esp32s3', '--port', a.port, *args], capture_output=True, text=True)
    if r.returncode:
        sys.exit((r.stdout + r.stderr)[-600:])
    return r.stdout


with tempfile.TemporaryDirectory() as d:
    f = os.path.join(d, 'head.bin')
    tool('--after', 'no-reset', 'read-flash', '0x8000', '0x8000', f)
    with open(f, 'rb') as h:
        head = h.read()

slots, ota = {}, None
for i in range(0, 0xC00, 32):
    e = head[i:i + 32]
    if e[:2] != b'\xaa\x50':
        break
    kind, sub, at, size = struct.unpack('<BBII', e[2:12])
    name = e[12:28].rstrip(b'\0').decode()
    if kind == 0 and 16 <= sub < 32:
        slots[sub - 16] = (name, at, size)
    if kind == 1 and sub == 0:
        ota = at - 0x8000

best = 0
if ota is not None:
    for k in (0, 0x1000):
        seq, state = struct.unpack('<I20xI', head[ota + k:ota + k + 28])
        if seq != 0xFFFFFFFF and state not in (3, 4):
            best = max(best, seq)
name, at, size = slots.get((best - 1) % len(slots), ('', 0, 0)) if best and slots else ('', 0, 0)
if not name.startswith('ommati'):
    names = [s for s in slots.values() if s[0].startswith('ommati')]
    if not names:
        sys.exit('No Ommatidion slot found. Install it once with Launcher first.')
    name, at, size = names[0]
if os.path.getsize(a.image) > size:
    sys.exit(f'The build does not fit: {os.path.getsize(a.image)} bytes, {size} available.')
print(f'{name} at {at:#x}')
print('\n'.join(l for l in tool('--baud', '921600', 'write-flash', hex(at), a.image).splitlines() if 'verified' in l or 'Wrote' in l))
