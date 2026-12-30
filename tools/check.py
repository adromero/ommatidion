import os
import re
import subprocess
import sys


from apps import index
from strip_comments import strip

BAD = {
    'local path': r'[A-Za-z]:[\\/]+(?:Users|Program Files)|/(?:home|Users)/\w+|AppData',
    'hardware address': r'\b(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}\b',
    'email': r'[\w.+-]+@(?!users\.noreply)[\w-]+\.(?:com|net|org|io)\b',
    'secret': r'gh[pousr]_\w{20,}|github_pat_\w+|-----BEGIN [A-Z ]*PRIVATE KEY|AKIA[0-9A-Z]{16}',
}
VENDOR = ('src/components/bhy2/', 'src/components/lua/')
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
listed = subprocess.run(['git', 'ls-files', '-co', '--exclude-standard'], cwd=root, capture_output=True, text=True, check=True)
extra = [x.strip() for x in open(os.path.join(root, 'notes', 'private-words.txt'), encoding='utf-8')] if os.path.exists(os.path.join(root, 'notes', 'private-words.txt')) else []
bad = 0
for name in sorted(set(listed.stdout.splitlines())):
    path = os.path.join(root, name)
    if not os.path.isfile(path):
        continue
    with open(path, 'rb') as f:
        raw = f.read()
    text = raw.decode('utf-8', 'replace')
    found = [k for k, p in BAD.items() if name != 'tools/check.py' and re.search(p, text)]
    found += ['private word'] if any(w and w.lower() in text.lower() for w in extra) else []
    if not name.startswith(VENDOR) and name.endswith(('.c', '.h')) and strip(text) != text.replace('\r\n', '\n'):
        found.append('comments')
    if len(raw) > 1500000:
        found.append('large file')
    for k in found:
        print(f'{name}: {k}')
        bad = 1
with open(os.path.join(root, "apps", "index.txt"), newline="") as f:
    if f.read() != index():
        print("apps/index.txt is out of date: run tools/apps.py")
        bad = 1
sys.exit(bad)
