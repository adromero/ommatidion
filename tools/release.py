import hashlib
import os
import re
import shutil

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
image = os.path.join(root, 'src', 'build', 'watch_os.bin')
with open(image, 'rb') as f:
    data = f.read()
with open(os.path.join(root, 'src', 'CMakeLists.txt')) as f:
    version = re.search(r'PROJECT_VER "([\d.]+)"', f.read()).group(1)
built = data[48:80].split(b'\0')[0].decode()
if built != version:
    raise SystemExit(f'The build is {built}, the source says {version}. Build again.')
if b'parts off: ' in data:
    raise SystemExit('This build contains the overnight test. Build without NIGHT_TEST.')
out = os.path.join(root, 'dist')
os.makedirs(out, exist_ok=True)
shutil.copyfile(image, os.path.join(out, 'ommatidion.bin'))
with open(os.path.join(out, 'latest.txt'), 'w', newline='\n') as f:
    f.write(f'{version} {len(data)} {hashlib.sha256(data).hexdigest()}\n')
print(version, len(data))
