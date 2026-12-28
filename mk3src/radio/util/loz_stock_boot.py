# SPDX-License-Identifier: GPL-2.0-or-later
"""Extract ONLY the v2.12.6 TX16SMK3 official 64 KiB boot region at build time.

No device access. Input is the published, byte-checked upstream .uf2.
The generated UF2 still writes the whole boot region (no app-only update).
"""
from pathlib import Path
import hashlib, struct, sys

source = Path(sys.argv[1])
dest = Path(sys.argv[2])
if source.stat().st_size != 3122176:
    raise ValueError('Expected official tx16smk3-d218bfe.uf2')
data = source.read_bytes()
if hashlib.sha256(data).hexdigest() != '3271eb1abb29bfcf6790cd2451511f38467fe59f63959a6724d6cc5e9cd51c8d':
    raise ValueError('Wrong stock image SHA256')
boot = bytearray()
for i in range(256):
    r = data[512*i:512*(i+1)]
    if struct.unpack_from('<6I',r,8) != (0x8000,0x08000000+256*i,256,i,6098,0) or b'tx16smk3' not in r[288:]:
        raise ValueError('Wrong board or boot layout')
    boot.extend(r[32:288])
if len(boot)!=65536 or hashlib.sha256(boot).hexdigest()!='fdf8f0e96a3ed9ac32813f3e6eb6914eec1593b990e54b02a983283e49ccd8bc':
    raise ValueError('Boot region changed')
dest.write_bytes(boot)
print('Embedded official TX16SMK3 v2.12.6 boot region',hashlib.sha256(boot).hexdigest())
