import hashlib
import hmac
import struct
import sys

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

PUBLIC = bytes.fromhex('8b3387e9c5cdea6ac9e5edbaa115cd72')


def packet(key, at, text, path=b''):
    plain = struct.pack('<IB', at, 0) + text.encode()
    plain += bytes(-len(plain) % 16)
    e = Cipher(algorithms.AES(key[:16]), modes.ECB()).encryptor()
    data = e.update(plain) + e.finalize()
    mac = hmac.new(key.ljust(32, b'\0'), data, hashlib.sha256).digest()[:2]
    return plain, bytes([0x15, len(path)]) + path + hashlib.sha256(key).digest()[:1] + mac + data


assert hashlib.sha256(b'#test').hexdigest().startswith('9cd8fcf22a47333b591d96a2b848b73f')
name = 'Ridge Relay'.encode()
advert = bytes([0x11, 2, 9, 8]) + bytes(range(1, 33)) + struct.pack('<I', 1767139200) + bytes(64) + bytes([0x92]) + struct.pack('<ii', 41882310, -87623450) + name
with open(sys.argv[1], 'w', newline='\n') as f:
    for key, at, text, path in ((PUBLIC, 1767139200, 'Mara: Good morning mesh', b''), (PUBLIC, 1767139201, 'Bo: ' + 'x' * 156, b'\x10\x20\x30')):
        plain, whole = packet(key, at, text, path)
        print('G', key.hex(), at, plain.hex(), whole.hex(), text, sep='\t', file=f)
    print('A', advert.hex(), sep='\t', file=f)
