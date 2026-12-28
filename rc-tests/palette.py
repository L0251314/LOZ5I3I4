"""Verify the default theme from displayed pixels, not just theme constants."""
from pathlib import Path
from collections import Counter
from PIL import Image
import json
if not __debug__:raise SystemExit('Enable assertions')
base=Path(__file__).resolve().parents[1]
build=base/'build'
def flow(key):
    return build/json.loads((build/('flow-'+key+'.json')).read_text(encoding='utf-8'))['work']
def rgb(c):
    return (c>>16,(c>>8)&255,c&255)
def near(a,b):
    return all(abs(x-y)<=8 for x,y in zip(a,rgb(b)))
images={}
def get(path):
    if path not in images:
        with Image.open(path) as raw:
            assert raw.size==(800,480)
            images[path]=Counter(dict((col,n) for n,col in raw.convert('RGB').getcolors(800*480)))
    return images[path]
log={}
def contains(path,hex,minn):
    actual=sum(n for color,n in get(path).items() if near(color,hex))
    assert actual>=minn,(path,format(hex,'06x'),minn,actual)
    log[path.stem+'-'+format(hex,'06x')]=actual
home=flow('pid')/'newhome.png'
for col,m in [(0x080b10,32000),(0xff642c,600),(0xed5319,3200),(0x151a22,40000)]:contains(home,col,m)
for i in ['FREESTYLE','RACING','WHOOP','CINEWHOOP']:
    contains(flow('airframes')/(i+'.png'),0xed5319,3200)
for tag,name in [('radio','sys'),('scripts','catalog'),('themes','restored'),('radio','classic')]:
    contains(flow(tag)/(name+'.png'),0xed5319,2980)
for tag,name,col in [('radio','quick',0xc64b17),('editors','modelEditor',0xff8a58),('editors','radioEditor',0xff8a58),
                     ('boot','off',0xff6b2c),('boot','boot',0xff642c)]:
    contains(flow(tag)/(name+'.png'),col,300)
for i,c in enumerate([0xff8a58,0x56e5cc,0x66c7ff,0xaca0ff,0xff93c6,0xff7867,0xffcf58,0xe7f0fa]):
    path=flow('themes')/('color'+str(i)+'.png')
    contains(path,0xed5319 if i==0 else c,9500)
for api in range(45,50):
    p=build/('tabs'+str(api))/'Pid_0.png'
    for c,m in [(0xffbb00,3340),(0x151515,38000),(0x42351b,4000),(0xe24761,110),(0x49c747,110),(0x477ac7,110)]:
        contains(p,c,m)
    contains(p.parent/'Linked.png',0xed5319,3200)
for p in images:
    assert sum(n for col,n in get(p).items() if near(col,0xc2f65b))<20,p
report=dict(frames=len(images),colors=8,bf_versions=5,default="classic orange",station="classic yellow",pixels=log)
(build/'colors.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('PASS',len(images),'frame palettes incl. all 8 themes and 5 BF versions')
