"""Independent UF2 checks for the TX16SMK3 and visual asset verification.
Run after building. No device access. Must not run with -O.
"""
from pathlib import Path
import json,sys,re,hashlib,struct
from elftools.elf.elffile import ELFFile

if not __debug__:
    sys.exit("Checks require normal Python, without -O")
root=Path(__file__).resolve().parents[1]
build=root/(sys.argv[1] if len(sys.argv)>1 else 'build/arm')
et=root/'mk3src'
loz=et/'radio/src/gui/colorlcd/loz'
uf=(build/'firmware.uf2').read_bytes()
assert len(uf)%512==0 and len(uf)>1024
count=len(uf)//512
tagDevice=0x650d9d
tagVersion=0x9fc7bc
tagBoot=0xe60835
reboot=0
devices=set()
versions=set()
chunks={}
for b in range(count):
    rec=uf[b*512:(b+1)*512]
    assert rec[:8]==b'UF2\n\x57\x51\x5d\x9e' and rec[-4:]==b'\x30\x6f\xb1\n',b
    flags,addr,size,no,n,device=struct.unpack_from('<6I',rec,8)
    assert no==b and n==count and flags in [0x8000,0x8001] and device==0,b
    pos=size+32
    tags={}
    while rec[pos]:
        length=rec[pos]
        assert 4<=length<=508-pos
        tag=int.from_bytes(rec[pos+1:pos+4],'little')
        assert tag not in tags
        tags[tag]=rec[pos+4:pos+length]
        pos+=(length+3)&~3
    assert not any(rec[pos:508])
    devices.add(tags[tagDevice])
    versions.add(tags[tagVersion])
    if flags&1:
        assert addr==0x2001fffc and size==4 and rec[32:36]==b'BDFU'
        assert tags[tagBoot]==b'\x00\x00\x00\x08'
        reboot+=1
        continue
    assert addr%256==0 and size==256 and addr not in chunks
    assert (0x08000000<=addr<0x08020000) or (0x90000000<=addr<0x90800000)
    chunks[addr]=rec[32:288]
assert reboot==1
assert devices=={b'tx16smk3'},devices
assert len(versions)==1 and b'loz5i3i4' in next(iter(versions)).lower(),versions
def in_file(addr,size):
    return b''.join(chunks[p] for p in range(addr&~255,addr+size,256))[addr%256:addr%256+size]

used=set()
length=0
with open(build/'firmware.elf','rb') as f:
    elf=ELFFile(f)
    assert elf['e_machine']=='EM_ARM'
    for seg in elf.iter_segments():
        if seg['p_type']!='PT_LOAD' or not seg['p_filesz']:continue
        addr=seg['p_paddr']
        size=seg['p_filesz']
        assert in_file(addr,size)==seg.data(),hex(addr)
        used.update(range(addr&~255,addr+size,256))
        length+=size
    assert used==chunks.keys()
    sym=elf.get_section_by_name('.symtab')
    symbols={s.name:s['st_value'] for s in sym.iter_symbols()}
    assert symbols['_heap_end']-symbols['_heap_start']>2*800*480*2
    assert not any('mockSelect' in n or 'mockSend' in n or 'mockOnline' in n or 'mockAir' in n or 'mockPower' in n for n in symbols)
    for s in ['3loz4Deck','3loz6splash','3loz9RadioPort','3loz6Reader','stationTx']:
        assert any(s in n for n in symbols),s

    assert elf.little_endian
    assert not any('LOZ_SIMULATOR_TEST' in n or 'mockSession' in n or 'saveReport' in n or 'localPreview' in n for n in symbols)
    heap=symbols['_heap_end']-symbols['_heap_start']
    stack=sym.get_symbol_by_name('menusStack')[0]['st_size']
    assert stack>=16384
    # Compare generated images, icon masks and fonts with linked contents.
    assetCount=0
    required={f'art_model{i}' for i in range(4)}|{f'art_mini{i}' for i in range(4)}|{'art_wake','art_word','art_crest','art_emblem','art_splash'}
    found=set()
    for path in (loz/'art.inc',loz/'glyphs.inc'):
        body=path.read_text(encoding="utf-8")
        for match in re.finditer(r'static const char ([a-zA-Z0-9_]+)\[\]=\s*([^;]+);',body):
            key=match[1]
            data=bytes.fromhex(''.join(re.findall(r'\\x([a-fA-F0-9]{2})',match[2])))
            syms=sym.get_symbol_by_name(f'_ZN3lozL{len(key)}{key}E')
            if not syms:continue  # linker strips unused art
            s=syms[0]
            assert s['st_size']==len(data)+1 and data,key
            section=elf.get_section(s['st_shndx'])
            offset=s['st_value']-section['sh_addr']
            # Avoid reading a multi-MiB section for every small icon.
            f.seek(section['sh_offset']+offset)
            assert f.read(len(data))==data,key
            found.add(key)
            assetCount+=1
    assert required<=found,required-found
    assert len([i for i in found if re.fullmatch('p[0-9]+',i)])>=12
    assert assetCount>210
internal=b''.join(chunks[k] for k in sorted(chunks) if k<0x08020000)
app=b''.join(chunks[k] for k in sorted(chunks) if 0x90000000<=k<0x90800000)
boot=(build/'bootloader.bin').read_bytes()
fw=(build/'firmware.bin').read_bytes()
assert len(internal)==65536 and len(boot)<=len(internal)
assert internal==boot.ljust(65536,b'\xff'),"Bootloader differs from its embedded copy; rebuild both targets"
assert 0<len(fw)<=len(app)<=8388608
assert app==fw.ljust(len(app),b'\xff'),"external flash payload mismatch"
assert b"LOZ5I3I4" in app
assert not any(x in app.lower() for x in (b':/users/',b':\\users\\',b'/home/',b'/users/')), 'private build path in image'
assert hashlib.sha256(internal).hexdigest()=='fdf8f0e96a3ed9ac32813f3e6eb6914eec1593b990e54b02a983283e49ccd8bc', 'unverified bootloader'
for marker in (b'LOZ5I3I4-VirtualSD',b'LOZ5I3I4 TEST',b'LOZ OVERFLOW',b'FLOW 5',b'APEX-MK3',b'LOZ_TEST_SPLASH'):
    assert marker not in app,marker
for marker in ('黑匣子','黑盒','blackbox','dataflash'):
    for ext in ('*.cpp','*.h','*.inl'):
        for src in loz.glob(ext):assert marker not in src.read_text(encoding='utf-8').lower(),src
result={'device':next(iter(devices)).decode(),'version':next(iter(versions)).decode(),
        'uf2_blocks':count,'reboot_tags':reboot,'ELF_load_bytes':length,
        'bootloader_bytes':len(boot),'internal_bytes':len(internal),'external_bytes':len(app),
        'external_spare':8388608-len(app),'heap_range_before_runtime':heap,'menu_stack_bytes':stack,
        'embedded_assets_checked':assetCount,'UF2_bytes':len(uf),'sha256':hashlib.sha256(uf).hexdigest()}
(build/'verification.json').write_text(json.dumps(result,indent=2)+'\n',encoding='ascii')
print(json.dumps(result))
