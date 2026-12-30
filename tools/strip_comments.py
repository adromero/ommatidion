import re
import sys

PATTERN = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|/\*.*?\*/|//(?:\\\n|[^\n])*', re.S)
KEEP = re.compile(r'copyright|licen[cs]e|keep:', re.I)


def strip(text):
    def swap(m):
        t = m.group(0)
        if t[0] != '/' or KEEP.search(t):
            return t
        return '\x00' + '\n' * t.count('\n')
    out = []
    for line in PATTERN.sub(swap, text.replace('\r\n', '\n')).split('\n'):
        had = '\x00' in line
        line = re.sub(r'[ \t]*\x00[ \t]*$', '', line).replace('\x00', ' ').rstrip()
        if line or not had:
            out.append(line)
    text = re.sub(r'\n{3,}', '\n\n', '\n'.join(out))
    return text.strip('\n') + '\n'


if __name__ == '__main__':
    check = sys.argv[1] == '--check'
    bad = 0
    for name in sys.argv[2 if check else 1:]:
        with open(name, encoding='utf-8', newline='') as f:
            old = f.read()
        new = strip(old)
        if check and new != old.replace('\r\n', '\n'):
            print('comments in', name)
            bad = 1
        elif not check:
            with open(name, 'w', encoding='utf-8', newline='\n') as f:
                f.write(new)
    sys.exit(bad)
