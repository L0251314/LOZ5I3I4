# Offline read-only checks for MK3 EdgeTX UF2 backup and update files.
from pathlib import Path
import argparse, re, json, struct, sys
from hashlib import sha256

def require(condition, description):
    if not condition: raise ValueError(description)

def inspect(path):
    p=Path(path)
    require(257*512 < p.stat().st_size <= 17 * 1024 * 1024, 'invalid container size')
    raw=p.read_bytes()
    require(len(raw)%512==0, 'partial last record')
    count=len(raw)//512
    versions=set()
    boot, app = bytearray(), bytearray()
    for i in range(count):
        r=raw[i*512:(i+1)*512]
        require(r[:8]==b'UF2\n\x57\x51\x5d\x9e' and r[508:]==b'\x30\x6f\xb1\n', f'magic {i}')
        flags,addr,size,no,n,family=struct.unpack_from('<6I',r,8)
        require(no==i and n==count and family==0, f'block header {i}')
        if i==256:
            require(flags==0x8001 and addr==0x2001fffc and size==4 and r[32:36]==b'BDFU', 'restart record')
        else:
            expected=0x08000000+256*i if i<256 else 0x90000000+256*(i-257)
            require(flags==0x8000 and size==256 and addr==expected, f'wrong address/flags {i}')
            (boot if i<256 else app).extend(r[32:288])
        tags={}
        offset=32+size
        while offset<508 and r[offset]:
            length=r[offset]
            require(4<=length<=508-offset, f'tag length {i}')
            tag=int.from_bytes(r[offset+1:offset+4],'little')
            require(tag not in tags, f'duplicate tag {i}')
            tags[tag]=r[offset+4:offset+length]
            offset+=(length+3)&~3
        require(tags.get(0x650d9d)==b'tx16smk3', f'wrong board {i}')
        require(0x9fc7bc in tags, f'no version {i}')
        versions.add(tags[0x9fc7bc].decode('ascii'))
        if i==256: require(tags.get(0xe60835)==struct.pack('<I',0x08000000),'restart tag')
    require(len(versions)==1, 'multiple versions')
    bsp,reset=struct.unpack_from('<II',boot)
    require(0x20000000<bsp<=0x20020000 and bsp%8==0, 'boot stack')
    require(0x08000000<reset<0x08010000 and reset&1, 'boot reset')
    require(b'Board-ID: tx16smk3' in boot,'wrong bootloader')
    sp,entry,length,vptr,sp2,entry2=struct.unpack_from('<6I',app)
    require(length>0 and (length+255)//256*256==len(app)<=8*1024*1024, 'invalid firmware length')
    require(sp==sp2 and sp%8==0 and 0x20000000<sp<=0x20020000, 'app stack')
    require(entry==entry2 and 0x90000000<entry<0x90000000+length and entry&1,'app entry')
    offset=vptr-0x90000000
    require(0<=offset<length,'version address')
    fversion=bytes(app[offset:offset+95]).split(b'\0')[0].decode('ascii')
    require(fversion=='edgetx-tx16smk3-'+next(iter(versions)).removeprefix('edgetx-'),'wrong app name/version')
    bootver=re.search(rb'UF2 Bootloader [^\x00\r\n]+',boot)
    require(bootver,'boot label')
    return dict(file=p.name,board='tx16smk3',version=fversion,bootloader=bootver.group().decode('ascii'),
                uf2_bytes=len(raw),uf2_blocks=count,app_bytes=length,sha256=sha256(raw).hexdigest(),
                internal_64KiB_sha256=sha256(boot).hexdigest(),external_padded_sha256=sha256(app).hexdigest())

if __name__=='__main__':
    ap=argparse.ArgumentParser(description='Offline UF2 read-only structural verification, no flashing')
    ap.add_argument('files',nargs='+')
    for f in ap.parse_args().files: print(json.dumps(inspect(f),indent=2))
